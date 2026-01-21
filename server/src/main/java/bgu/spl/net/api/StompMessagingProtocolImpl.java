package bgu.spl.net.api;
import java.lang.String;
import java.util.concurrent.ConcurrentHashMap;
import bgu.spl.net.impl.data.Database;
import bgu.spl.net.impl.data.LoginStatus;
import bgu.spl.net.srv.Connections;


public class StompMessagingProtocolImpl implements StompMessagingProtocol<String>
{   private int connectionId;
    private Connections<String> connections;
    private boolean shouldTerminate = false;
    ConcurrentHashMap<String, String> lineByLine = new ConcurrentHashMap<>();
    ConcurrentHashMap<Integer, String> channels; 

    
    @Override
    public void start(int connectionId, Connections<String> connections) 
    {
        this.connectionId = connectionId;
        this.connections = connections;
        channels = new ConcurrentHashMap<>();
    }

    @Override
    public void process(String message) 
    {   
        lineByLine.clear();
        String command = getCommand(message);
        readLineByLine(message.substring(message.indexOf("\n")));
        switch (command) {
            case Commands.ClientCommands.CONNECT:
                handleConnect();
                break;
            case Commands.ClientCommands.SEND:
                handleSend(message);
                break;
            case Commands.ClientCommands.SUBSCRIBE:
                handleSubscribe();
                break;
            case Commands.ClientCommands.UNSUBSCRIBE:
                handleUnsubscribe();
                break;
            case Commands.ClientCommands.DISCONNECT:
                handleDisconnect();
                break;
            default:
                break;
        }

    }

    private void readLineByLine(String message) 
    {
    String[] lines = message.split("\n");
    for(String line : lines)
    {   
        
        if(line.isEmpty() || line.equals("\r")) continue;
        
        int colonIndex = line.indexOf(':');
        if(colonIndex != -1)
        {
            String key = line.substring(0, colonIndex).trim(); 
            String val = line.substring(colonIndex + 1).trim();
            lineByLine.putIfAbsent(key, val);
        }
    }

    }

    private String getCommand(String message) 
    {
        return message.substring(0, message.indexOf("\n")).trim();
    }

    @Override
    public boolean shouldTerminate() 
    {   
        return shouldTerminate;
    }

    private void handleConnect()
    {
        String toSend = "";
        String username = lineByLine.get("login");
        String password = lineByLine.get("passcode");
        LoginStatus status = Database.getInstance().login(connectionId, username, password);
        String receiptId = lineByLine.get("receipt");
        
        if (username == null || password == null) {
        String error = buildErrorMsg("CONNECT frame: missing login or passcode", receiptId);
        connections.send(connectionId, error);
        shouldTerminate = true; 
        return;
        }

        if(status == LoginStatus.ADDED_NEW_USER || 
            status == LoginStatus.LOGGED_IN_SUCCESSFULLY)
        {
            toSend += Commands.ServerCommands.CONNECTED + "\n";
            toSend += "version:1.2\n\n" + "\u0000";
        }
        else
        {   
            if(status == LoginStatus.WRONG_PASSWORD)
                toSend = buildErrorMsg("Wrong password", receiptId);
            else if(status == LoginStatus.ALREADY_LOGGED_IN)
                toSend = buildErrorMsg("User already logged in", receiptId);  
            else toSend = buildErrorMsg("already connected", receiptId);
            shouldTerminate = true;
            receiptId = null;
        }
        connections.send(connectionId, toSend);
        sendReceipt(receiptId);
    }
    
    private void handleSend(String msg)
    {   String channelName = lineByLine.get("destination"); 
        String receiptId = lineByLine.get("receipt"); 
        String fileName = lineByLine.get("filename");
        if(!channels.containsValue(channelName))
        {   
            connections.send(connectionId, buildErrorMsg("This client is not subscribed to channel:" + channelName, receiptId));
            receiptId = null;
            shouldTerminate = true;
        }
        else 
        {
            try 
            {   
                String message = extractBodyMsg(msg);
                if(fileName != null)
                    Database.getInstance().trackFileUpload(Database.getInstance().getUserName(connectionId),fileName , channelName);
                
                connections.send(channelName, message);
                sendReceipt(receiptId);
                
            } catch (Exception e) 
            {   shouldTerminate = true;
                connections.send(connectionId, buildErrorMsg(e.getMessage(), receiptId));
            }
            
        }
    }

    

    private String extractBodyMsg(String message) 
    {
        int blankLineIndex = message.indexOf("\n\n");
        int separatorLength = 2;

        if (blankLineIndex == -1) 
        {
            blankLineIndex = message.indexOf("\r\n\r\n");
            separatorLength = 4;
        }
        if (blankLineIndex == -1) 
            return "";

        int bodyStart = blankLineIndex + separatorLength;
        int nullPos = message.indexOf('\u0000', bodyStart);
        if (nullPos != -1) return message.substring(bodyStart, nullPos);
        else return message.substring(bodyStart);


    }

    private void handleSubscribe()
    {
        String dst = lineByLine.get("destination");
        String id = lineByLine.get("id");
        String receiptId = lineByLine.get("receipt"); 

        try 
        {
            connections.subscribe(dst, Integer.valueOf(id), connectionId);
            channels.put(Integer.valueOf(id), dst);
            sendReceipt(receiptId); 
        } 
        catch (Exception e) 
        {
            shouldTerminate = true;
            connections.send(connectionId, buildErrorMsg(e.getMessage(), receiptId));
        }
        
    }
    private void handleUnsubscribe()
    {
        String id = lineByLine.get("id");
        String receiptId = lineByLine.get("receipt"); 
        try 
        {
            if(!channels.containsKey(Integer.valueOf(id))) throw new IllegalArgumentException("Check subscription id please.");
            String channelName = channels.get(Integer.valueOf(id)); 
            connections.unsubscribe(channelName, connectionId);
            channels.remove(Integer.valueOf(id));

            sendReceipt(receiptId); 
        } 
        catch (Exception e) 
        {
            shouldTerminate = true;
            connections.send(connectionId, buildErrorMsg(e.getMessage(), receiptId));
        }
    }
    private void handleDisconnect()
    {
        String receiptId = lineByLine.get("receipt"); 
        try 
        {   
            sendReceipt(receiptId);
            connections.disconnect(connectionId);
            shouldTerminate = true;
        } 
        catch (Exception e) 
        {
            shouldTerminate = true;
            connections.send(connectionId, buildErrorMsg(e.getMessage(), receiptId));
        }
    }

    private String buildErrorMsg(String msg, String receiptId)
    {
        String errorMsg = Commands.ServerCommands.ERROR+"\n";
        if(receiptId != null) errorMsg+="receipt-id:" + receiptId + "\n";
        errorMsg += "message:" + msg;
        errorMsg += "\n\n\u0000";
        return errorMsg;
    }
    private void sendReceipt(String receiptId)
    {   
        if(receiptId != null)
        {
            String toSend = Commands.ServerCommands.RECEIPT +"\nreceipt-id:"+ receiptId;
            toSend+="\n\n\u0000";
            connections.send(connectionId, toSend);
        }
    }
}
